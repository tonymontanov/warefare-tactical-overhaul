function generate_post(title, poster, message, link, full, comments)
{
	var link_text = CommentsLink + '(' + comments + ')';
	var add_text = "";

	if (comments == 0)
	{
		link_text = CommentsLink;
	}

	if (full == true) 
	{
		link_text = BackLink;
	}
	else
	{
		add_text = "..";
	}
	//функция вывода поста в хтмл
	//использует форматирование заданное в ксс
	d.write('<div class="post">');
	d.write('<div class="postheader">');
	//выводим заголовок поста
	d.write('<a href="' + link + '" target="_self" class="title">');
	d.write('<span class="h2">' + title + '</span><br>');
	d.write('</a>');
	//выводим подзаголовок - автора поста и время с датой
	d.write('<span class="plaintext">' + poster + '</span>');
	d.write('</div>');
	d.write('<div class="postbody">');
	//выводим текст
	d.write(message + add_text);
	d.write('</div>');
	d.write('<div class="postbottom">');
	//добавляем ссылку на полный пост
	//if (link != "#")
	//{
		d.write('<a href="' + link + '" target="_self" class="link">' + link_text + '</a>');
	//}
	//else
	//{
	//	d.write('<a href="#" target="_self">' + link_text + '</a>');
	//}
	d.write('</div>');
	d.write('</div>');
};

function generate_comment(title, poster, message)
{
	var url_str = "#top";//window.location;
	//функция вывода поста в хтмл
	//использует форматирование заданное в ксс
	d.write('<div class="post">');
	d.write('<div class="commentheader" align="left">');
	//выводим заголовок поста
	d.write('<span class="h3">' + title + '</span><br>');
	//выводим подзаголовок - автора поста и время с датой
	d.write('<span class="plaintext">' + poster + '</span>');
	d.write('</div>');
	d.write('<div class="commentbody">');
	//выводим краткий текст
	d.write(message);
	d.write('</div>');
	d.write('<div class="commentbottom">');
	//добавляем ссылку на полный пост
	d.write('<a href="'+url_str+'" target="_self" class="link">' + UpLink + '</a>');
	d.write('</div>');
	d.write('</div>');
};

function generate_update(title, link, comments)
{
	var link_text = title + '&nbsp;(' + comments + ')&nbsp;>>';

	if (comments == 0)
	{
		link_text = title + '&nbsp;>>';
	}
	
	d.write('<div class="updatebody">');
	//выводим краткий текст
	d.write('<a href="' + link + '" target="_self" class="link">' + link_text + '</a>');
	d.write('</div>');
};

function generate_updatepanel(title, link, start, comments)
{
	var link_text = title + '&nbsp;(' + comments + ')';
	
	if (comments == 0)
	{
		link_text = title;
	}

	if (start == true)
	{
		d.write('<span class="updatepanelbodystart">');
	}
	else
	{
		d.write('<span class="updatepanelbody">');
	}
	//выводим краткий текст
	d.write('<a href="' + link + '" target="_self" class="link">' + link_text + '</a>');
	d.write('</span>');
};
